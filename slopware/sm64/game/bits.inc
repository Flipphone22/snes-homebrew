/* What flies about: splinters, stars, sparkles, dust, drops, bubbles, leaves: part of objects.c. The numbers are the decomp's (break_particles, collide_particles,
   ground_particles, white_puff, coin, sparkle_spawn, pyramid_top .inc.c), but fewer at once. Two heaps: what Mario stirs up, and all else; each is one thing for the painter */
struct Bit { s16 x, y, z, vx, vy, vz; u8 kind, t; u16 size; };
#define BITS 24                 /* the first half: others', the second: his */
#ifdef ON_PC
static struct Bit sBit[BITS];
#else
#define sBit ((struct Bit *) 0x417E00)      /* behind Mario's rows of the second picture: snes/main.s, m_spans */
#endif
static u16 sBitsIn[2];           /* which places are taken, a bit for each */
static u8 sBitAt[2], sBitsOn;   /* whose place the next one gets; steps until all are over */
enum { B_CHUNK = 1, B_SPLINTER, B_STARS, B_SPARK = B_STARS + 5, B_COINSPARK, B_FLAKE, B_LEAF, B_BUBBLE, B_SPLASH, B_TRIANGLE, B_DUST, B_MIST, B_PIECE, B_DROP, B_SHELLFIRE, B_WIND, B_GLINT, B_COIN, B_NUMBER, B_BIRD, B_BLAST, B_LAVA, B_LAVABUBBLE, B_RING, B_SMOKE, B_PANT, B_DEATH, B_GUST, B_BLACK, B_BIGBLAST, B_BURNT, B_WAVE, B_PURPLE, B_BURST, B_FOAM, B_DROPS, B_SAND, B_KINDS };
/* its first picture, how many, how long each; life; how it falls; how its size goes on, of 256, each step */
static const struct { u16 shape; u8 n, per, life; s8 falls, grows; } kBit[B_KINDS] = {
    { 0 }, { SHAPE_CHUNK, 2, 2, 18, 0, 0 }, { SHAPE_SPLINTER, 2, 2, 18, 0, 0 }, { SHAPE_STARS, 1, 1, 18, 0, 0 }, { SHAPE_STARS + 1, 1, 1, 18, 0, 0 }, { SHAPE_STARS + 2, 1, 1, 18, 0, 0 }, { SHAPE_STARS + 3, 1, 1, 18, 0, 0 },
    { SHAPE_STARS + 4, 1, 1, 10, 0, -14 }, { SHAPE_SPARK, 5, 2, 9, 0, 0 }, { SHAPE_COINSPARK, 4, 2, 8, 0, 0 }, { SHAPE_WHITE, 1, 1, 14, 4, 0 }, { SHAPE_LEAF, 1, 1, 60, 1, 0 }, { SHAPE_BUBBLE, 1, 1, 40, 0, 0 },
    { SHAPE_SPLASH, 4, 4, 16, 0, 0 }, { SHAPE_TRIANGLE, 1, 1, 6, 0, -40 }, { SHAPE_MIST, 1, 1, 5, 0, 0 }, { SHAPE_MIST, 1, 1, 12, 4, 0 }, { SHAPE_CHUNK, 2, 2, 60, 2, 0 }, { SHAPE_WHITE, 1, 1, 12, 4, 0 }, { SHAPE_FLAME, 1, 1, 11, 4, -19 },
    { SHAPE_WHITE, 1, 1, 15, 0, 0 }, { SHAPE_SPARK, 5, 2, 9, 0, 0 }, { SHAPE_COIN, 1, 1, 18, 0, 0 }, { SHAPE_NUMBER - 1, 1, 1, 36, 0, 0 }, { SHAPE_BIRD, 1, 1, 120, 0, 0 }, { SHAPE_BLAST, 4, 2, 8, 0, 28 }, { SHAPE_FLAME, 1, 1, 36, 4, 0 }, { SHAPE_LAVABUBBLE, 8, 2, 16, 0, 0 },
    /* the white clouds: cloud() */ { SHAPE_MIST, 1, 1, 20, 0, 0 }, { SHAPE_SMOKE, 2, 4, 7, 0, 0 }, { SHAPE_MIST, 1, 1, 6, 0, 0 }, { SHAPE_SMOKE, 2, 5, 10, 0, 0 }, { SHAPE_MIST, 1, 1, 15, 0, 0 }, { SHAPE_BLACK, 1, 1, 8, 0, 0 }, { SHAPE_BLAST, 4, 7, 28, 0, 0 }, { SHAPE_BLACK, 1, 1, 24, 0, 0 },
    { SHAPE_WAVES, 4, 2, 16, 0, 0 }, { SHAPE_MARBLE, 1, 1, 10, 0, 0 }, { SHAPE_BUBBLE, 1, 1, 10, 0, 0 }, { SHAPE_WHITE, 1, 1, 50, 0, 0 }, { SHAPE_DROPS, 6, 1, 6, 0, 0 }, { SHAPE_SAND, 1, 1, 15, 0, 0 } };
static u16 sBurns;              /* the step in which he was on fire last */
static u16 sIdles;              /* the step in which he lay still in the water last */
static u16 sWild;
/* outside DETAIL: FANCY about half as many of all that flies about: each costs as much as a small polygon */
static u8 fewer(u8 n) { return render_fancy ? n : (n + 1) >> 1; }
static u16 wild(void) { sWild = sWild * 5 + 0x3619; return sWild ^ sWild >> 7; }
static s16 about(u8 n) { return (s16) ((u16) (wild() & 255) * n >> 8) - (n >> 1); }     /* - n / 2 to n / 2 */
static struct Bit *bit(u8 his, u8 kind, s16 x, s16 y, s16 z, s16 vx, s16 vy, s16 vz, u16 size) {
    struct Bit *b = &sBit[sBitAt[his]];
    if (!sBitsOn) sBitsIn[0] = sBitsIn[1] = 0;
    sBitsIn[his] |= 1 << (sBitAt[his] - (his ? BITS / 2 : 0));
    if (++sBitAt[his] == (his ? BITS : BITS / 2)) sBitAt[his] = his ? BITS / 2 : 0;
    b->x = x; b->y = y; b->z = z; b->vx = vx; b->vy = vy; b->vz = vz; b->kind = kind; b->t = 0; b->size = size;
    if (kBit[kind].life >= sBitsOn) sBitsOn = kBit[kind].life + 1;
    return b;
}
/* spawn_mist_particles_variable: size 46 is the usual one, a tenth of it is how large they are; 20 there */
static NOINLINE void puffs(s16 x, s16 y, s16 z, u16 size) {
    u8 i;
    u16 a = wild(), s = size * 51 >> 1;
    for (i = fewer(7); i; i--, a += render_fancy ? 0x2700 : 0x4000) bit(0, B_MIST, x, y, z, q15(42, sine(a)), 40 + about(20), q15(42, cosine(a)), s);
}
static NOINLINE void ring(u8 his, s16 x, s16 y, s16 z) { /* spawn_mist_from_global: along the ground, growing */
    u8 i;
    for (i = 0; i < 8; i += render_fancy ? 1 : 2) { u16 a = (i << 13) + (wild() & 0xFFF); bit(his, B_RING, x, y + 20, z, q15(13, sine(a)), 0, q15(13, cosine(a)), 768); }
}
#define smoke(x, y, z, size) bit(0, B_SMOKE, x, (y) + ((size) >> 3), z, 0, 0, 0, size)      /* bhvWhitePuffSmoke2, bhvSmoke; 256: as large as it is */
static void death_smoke(s16 x, s16 y, s16 z) { bit(0, B_DEATH, x, y + 20, z, 0, 0, 0, 2560); }      /* bhvBobombBullyDeathSmoke: ten times as large, 300 lower */
static void blast(s16 x, s16 y, s16 z) { bit(0, B_BLAST, x, y, z, 0, 0, 0, 512); }       /* bhvExplosion */
static void puff(s16 x, s16 y, s16 z) { puffs(x, y, z, 46); }
/* n to all sides at that speed, up at up - n / 2 to up + n / 2 */
static NOINLINE void bits(u8 kind, u8 n, s16 x, s16 y, s16 z, s16 speed, s16 up, u8 more, u16 size) {
    for (n = fewer(n); n; n--) { u16 a = wild(); bit(0, kind, x, y, z, q15(speed, sine(a)), up + about(more), q15(speed, cosine(a)), size); }
}
#define breaks(x, y, z) bits(B_SPLINTER, 10, x, (y) + 100, z, 30, 0, 50, 768)       /* spawn_triangle_break_particles(20 or 30, DIRT, 3, 4) */
#define snows(n, x, y, z, speed, up, size) bits(B_FLAKE, n, x, y, z, speed, up, 10, size)     /* mr_blizzard_spawn_white_particles */
#define breaks_small(x, y, z) bits(B_CHUNK, 9, x, (y) + 100, z, 30, 0, 50, 179)     /* (20, DIRT, .7, 3) */
static NOINLINE void coin_sparkles(s16 x, s16 y, s16 z) { u8 i; for (i = 0; i < 2; i++) bit(0, B_COINSPARK, x + about(60), y + about(60) + 25, z + about(60), 0, 0, 0, 256); }
static NOINLINE void number(u8 n, s16 x, s16 y, s16 z) { bit(0, B_NUMBER, x, y, z, n, 26, 0, 256); }
static void sparkle(s16 x, s16 y, s16 z) { bit(0, B_GLINT, x + about(90), y + about(90), z + about(90), 0, 0, 0, 256); }

static NOINLINE void purples(s16 x, s16 y, s16 z) { u8 i; for (i = fewer(10); i; i--) bits(B_PURPLE, 1, x, y, z, 20 + (wild() & 15), 30, 20, 256); }     /* bhvPurpleParticle */
/* wave_trail: foam on the water, every other step */
static NOINLINE void wake(s16 x, s16 z, u16 size) { if ((sTime & (render_fancy ? 1 : 3)) == 1) bit(0, B_WAVE, x, gMarioState->waterLevel + 5, z, 0, 0, 0, size); }
/* that he rides, koopa_shell.inc.c: on the water waves and drops, on lava flames, else it glitters */
static NOINLINE void shell_bits(struct MarioState *m) {
    s16 up = my - WHOLE(m->floorHeight);
    if (mag(my - m->waterLevel) < 10) {
        wake(mx, mz, 256);
        if (sTime & 1 && RAW(m->forwardVel) > 10L << 16) bit(1, B_DROP, mx + about(110), my, mz + about(110), 0, wild() & 31, 0, 150);
    } else if (mag(up) < 5 && m->floor && m->floor->type == SURFACE_BURNING) bit(1, B_SHELLFIRE, mx + about(110), my, mz + about(110), 0, wild() & 31, 0, 146);
    else if (render_fancy || sTime & 1) bit(1, B_GLINT, mx + about(90), my + 10 + about(90), mz + about(90), 0, 0, 0, 256);
}
/* envfx_bubbles.c: 15 on the lava within 3000 of him, 18 steps each. Only those that the camera can see are begun */
static NOINLINE void lava_bubbles(void) {
    s16 x = (wild() & 255) * 23 - 3000, z = (wild() & 255) * 23 - 3000, ahead, side;
    u16 yaw = gView.yaw;
    struct Surface *s;
    f32 h;
    if (!(wild() & 15)) sound_on(SND_QUIET_BUBBLE2, 120);
    ahead = q15(z, cosine(yaw)) + q15(x, sine(yaw)); side = mag(q15(x, cosine(yaw)) - q15(z, sine(yaw)));
    if (ahead < -600 || side > (ahead >> 1) + 900 || (sBitsOn && sBitsIn[0] >> sBitAt[0] & 1)) return;
    x += mx; z += mz;
    h = find_floor(x, my + 500, z, &s);
    if (s && s->type == SURFACE_BURNING) bit(0, B_LAVABUBBLE, x, WHOLE(h), z, 0, 0, 0, 256);
}
static NOINLINE u8 bit_goes(struct Bit *b) { /* a step; 0: it is over */
    if (b->kind == B_NUMBER) { /* orange_number.inc.c: hops; vx: which */
        b->y += b->vy; b->vy -= 2; if (b->vy < -21) b->vy = 14;
        if (++b->t >= 36) { b->kind = B_COINSPARK; b->t = 0; b->vx = b->vy = 0; b->y -= 30; if (sBitsOn < 9) sBitsOn = 9; }
        return 1;
    }
    b->x += b->vx; b->y += b->vy; b->z += b->vz;
    b->vy -= kBit[b->kind].falls;
    if (b->kind == B_LEAF) { if (b->vy < -5) b->vy = -5; b->vx = about(9); b->vz = about(9); }
    else if (b->kind == B_BUBBLE) { b->x += about(5); b->z += about(5); if (b->vy > 0 && b->y > gMarioState->waterLevel) b->t = 60; }
    else if (b->kind == B_MIST || b->kind == B_RING) { b->vx -= b->vx >> 4; b->vz -= b->vz >> 4; }
    else if (b->kind == B_DROP && b->vy < 0 && b->y < gMarioState->waterLevel) { b->kind = B_DROPS; b->t = 0; b->vx = b->vy = b->vz = 0; b->y = gMarioState->waterLevel + 5; b->size = 384 + (wild() & 255); if (sBitsOn < 7) sBitsOn = 7; return 1; }
    else if (b->kind == B_SAND) { u16 a = b->size + b->t * 0x3700; s16 v = 15 * b->t; b->vx = q15(v, sine(a)); b->vz = q15(v, cosine(a)); }      /* tweester_sand_particle: round and out; size: where to at first */
    else if (b->kind == B_FOAM && b->y > gMarioState->waterLevel) b->t = 60;
    else if (b->kind == B_SHELLFIRE && b->y < WHOLE(gMarioState->floorHeight)) b->t = 60;
    if (++b->t < kBit[b->kind].life) return 1;
    if (b->kind == B_BLAST && gMarioState->waterLevel > b->y) { u8 i; for (i = fewer(8); i; i--) bit(0, B_FOAM, b->x + about(100), b->y + about(100), b->z + about(100), 0, 4 + (wild() & 3), 0, 200); }     /* bhvBobombExplosionBubble, 40 there */
    b->kind = 0;
    return 0;
}
static NOINLINE void bits_step(void) {
    u8 his;
    struct Bit *b;
    if ((gLevel == 7 || gLevel == 25) && (wild() & 7) < (render_fancy ? 7 : 3)) lava_bubbles();
    if (!sBitsOn) return;
    sBitsOn--;
    for (his = 0; his < 2; his++) {
        u16 in = sBitsIn[his], one = 1;
        for (b = &sBit[his ? BITS / 2 : 0]; in; in >>= 1, one <<= 1, b++) if (in & 1 && !bit_goes(b)) sBitsIn[his] &= ~one;
    }
}
/* what his own doings stir up: m->particleFlags */
static const s8 kWallStars[7][2] = { { -32, 0 }, { 0, 0 }, { 32, 0 }, { -22, 22 }, { 22, 22 }, { -22, -22 }, { 22, -22 } }, kPunch[6][2] = { { -48, 0 }, { 48, 0 }, { -34, 34 }, { 34, 34 }, { -34, -34 }, { 34, -34 } };
static NOINLINE void bits_of_his(struct MarioState *m) {
    u32 f = m->particleFlags;
    u16 low = f;
    u8 i;
    u16 yaw = m->faceAngle[1];
    if (!f) return;
    if (low & PARTICLE_DUST) { if (sTime & 1) bit(1, B_DUST, mx + about(40), my + 30, mz + about(40), 0, 0, 0, 256); else if (render_fancy || !(sTime & 3)) bit(1, B_SMOKE, mx + about(40), my + 32, mz + about(40), 0, 0, 0, 256); }     /* each in every step, there */
    if (low & PARTICLE_VERTICAL_STAR || f & PARTICLE_TRIANGLE) {
        u8 stars = low & PARTICLE_VERTICAL_STAR ? 7 : 6;
        s16 ahead = stars == 7 ? 110 : 100, x = mx + q15(ahead, sine(yaw)), z = mz + q15(ahead, cosine(yaw));
        for (i = 0; i < stars; i++) {
            const s8 *k = stars == 7 ? kWallStars[i] : kPunch[i];
            u16 a = yaw + 0x8000 + ((u16) (u8) k[0] << 8), up = (u16) (u8) k[1] << 8;
            s16 v = q15(25, cosine(up));
            if (stars == 7 && !render_fancy && !(0x4D >> i & 1)) continue;
            bit(1, stars == 7 ? B_SPARK - 1 : B_TRIANGLE, x, my + (stars == 7 ? 30 : 60), z, q15(v, sine(a)), q15(25, sine(up)), q15(v, cosine(a)), stars == 7 ? 72 : 328);
        }
    }
    if (low & PARTICLE_HORIZONTAL_STAR) for (i = 0; i < 8; i += render_fancy ? 1 : 2) bit(1, B_SPARK - 1, mx, my - 20, mz, q15(25, sine(i << 13)), 14, q15(25, cosine(i << 13)), 72);
    if (f & PARTICLE_MIST_CIRCLE) ring(1, mx, my, mz);
    if (low & PARTICLE_SPARKLES) bit(1, B_COINSPARK, mx + about(100), my + 25 + about(100), mz + about(100), 0, 0, 0, 256);
    if (low & (PARTICLE_WATER_SPLASH | PARTICLE_SHALLOW_WATER_SPLASH)) {
        u8 deep = (low & PARTICLE_WATER_SPLASH) != 0;
        s16 y = deep ? gMarioState->waterLevel : my;
        if (deep) bit(1, B_SPLASH, mx, y, mz, 0, 0, 0, 256);
        for (i = fewer(deep ? 6 : 3); i; i--) { u16 a = wild(); bit(1, B_DROP, mx, y, mz, q15(deep ? 9 : 5, sine(a)), (deep ? 30 : 16) + about(16), q15(deep ? 9 : 5, cosine(a)), 100); }
    }
    if (low & PARTICLE_SHALLOW_WATER_WAVE) for (i = fewer(2); i; i--) { u16 a = yaw + 0x5000 + (u16) (wild() & 255) * 96; s16 v = 2 + (wild() & 7); bit(1, B_DROP, mx, my, mz, q15(v, sine(a)), 10 + (wild() & 7), q15(v, cosine(a)), 50 + (wild() & 63)); }
    if (low & PARTICLE_WAVE_TRAIL) wake(mx, mz, 256);
    if (low & PARTICLE_IDLE_WATER_WAVE) { sIdles = sTime; if (!sBitsOn) { sBitsIn[0] = sBitsIn[1] = 0; sBitsOn = 1; } }
    if (low & PARTICLE_BUBBLE && !(sTime & (render_fancy ? 7 : 15))) bit(1, B_BUBBLE, mx + about(100), my + 40, mz + about(100), 0, 7, 0, 256);
    if (low & PARTICLE_PLUNGE_BUBBLE && !(sTime & (render_fancy ? 1 : 3))) bit(1, B_BUBBLE, mx + about(150), my + about(150), mz + about(150), 0, 5, 0, 256);
    if (low & PARTICLE_FIRE) { /* flame_mario.inc.c: one flame, twice as large, at his seat (bits_drawn); every other step smoke, 24 steps long */
        sBurns = sTime;
        if ((sTime & (render_fancy ? 1 : 3)) == 1) { u16 a = yaw + 0x7000 + (wild() & 0x1FFF); bit(1, B_BURNT, mx - q15(30, sine(yaw)), my + 50, mz - q15(30, cosine(yaw)), q15(3, sine(a)), 8, q15(3, cosine(a)), 256); }
    }
    if (low & PARTICLE_LEAF) bit(1, B_LEAF, mx + about(80), my + 80, mz + about(80), 0, 2, 0, 512);
    if (low & (PARTICLE_DIRT | PARTICLE_SNOW)) for (i = fewer(2); i; i--) { u16 a = wild(); bit(1, low & PARTICLE_SNOW ? B_FLAKE : B_PIECE, mx, my, mz, q15(10, sine(a)), 20, q15(10, cosine(a)), low & PARTICLE_SNOW ? 70 : 32); }
    if (f & PARTICLE_BREATH) bit(1, B_PANT, mx, my + 62, mz, q15(20, sine(yaw)), -8, q15(20, cosine(yaw)), 256);
}
static s16 cloud(u8 k, s16 t) { /* how large, of 256, and how thick it is */
    s16 o = 100, grow = 256;
    if (k == B_MIST) { o = 254 - 21 * t; grow = 256 - 21 * t; }                 /* bhv_white_puff_exploding_loop */
    else if (k == B_RING) { o = 254 - 13 * t; grow = 13 * t + 13; }
    else if (k == B_DUST) { o = 50; grow = 26 + (t << 7); }                     /* bhv_white_puff_1_loop */
    else if (k == B_PANT) { o = 254 - 42 * t; grow = 128 + 42 * t; }          /* bhv_water_mist_loop */
    else if (k == B_BIGBLAST) { o = 255; grow = 256 + 164 * t; }                /* bhv_bowser_bomb_explosion_loop */
    seen_through(o);
    return grow;
}
static NOINLINE void waves(u8 on) { /* they lie on the water: as low as they look from here. The pictures are from 14 degrees above */
    s16 low;
    if (!on) { render_low = 256; render_fade = 0; return; }
    low = mag(sine(gView.pitch)) >> 5; render_low = low < 40 ? 40 : low; render_fade = 0;     /* all lines: a ring is often only four high */
}
static NOINLINE void bits_drawn(void) {
    u8 i;
    s16 x = 0, y = 0, z = 0, first = 1;
    const struct Bit *b;
    if (!sBitsOn) return;
    if (sIdles == sTime) { /* bhvIdleWaterWave; behind him, so that he is seen in it */
        u8 k = sTime >> 3 & 7;
        waves(1); render_speck(mx, gMarioState->waterLevel + 5, mz, SHAPE_WAVES + (k < 4 ? k : 6 - k & 3), 256); waves(0);
        render_cloud(mx - q15(60, sine(gView.yaw)), my, mz - q15(60, cosine(gView.yaw)));
    }
    for (i = 0; i < 2; i++, first = 1) {
      u16 in = sBitsIn[i];
      for (b = &sBit[i ? BITS / 2 : 0]; in; in >>= 1, b++) {
        if (!(in & 1)) continue;
        if (first) { x = b->x; y = b->y; z = b->z; first = 0; }
        { u8 k = b->kind, per = kBit[k].per, n = per == 1 ? b->t : per == 2 ? b->t >> 1 : per == 4 ? b->t >> 2 : b->t / per; s16 grow = 256 + kBit[k].grows * b->t; if (grow < 40) grow = 40; if (k == B_WAVE) { if (n > 3) { n = 3; grow = 453 - 25 * b->t; } waves(1); render_fade = 0x8000; } else if (k == B_DROPS) { waves(1); render_fade = 0; } else while (n >= kBit[k].n) n -= kBit[k].n; if (k == B_NUMBER) n = b->vx; if (k == B_MIST || k == B_DUST || (k >= B_RING && k <= B_BURNT)) grow = cloud(k, b->t); { u16 size = b->size; if (k == B_SAND) size = 256 + (wild() & 255);  render_speck(b->x, b->y, b->z, kBit[k].shape + n, mul_8(size, grow)); } render_fade = 0; if (k == B_WAVE || k == B_DROPS) waves(0); }
      }
      if (i && sBurns == sTime) {
        s16 yaw = gMarioState->faceAngle[1];
        s16 fx = mx - q15(30, sine(yaw)), fz = mz - q15(30, cosine(yaw));
        if (first) { x = fx; y = my + 47; z = fz; first = 0; }
        render_speck(fx, my + 47, fz, render_flames[0], 73);      /* the picture is seven times as large as the thing */
      }
      if (!first) render_cloud(x, y, z);
    }
}
