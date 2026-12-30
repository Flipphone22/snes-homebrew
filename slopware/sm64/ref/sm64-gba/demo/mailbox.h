/*
 * The mailbox: one frame of the game's state, handed to a console that only
 * draws it (the "ladder": the game runs somewhere else, each console draws
 * the same moment). Shared by the GBA ROMs and by the emulator runner.
 *
 * It lives at a fixed address near the top of work RAM. Two roles:
 *   MAIL_ROLE_SOURCE  the full demo (physics on the GBA) writes the state of
 *                     every frame it has just shown, when run in an emulator
 *                     with debug output on. Used to record a state stream.
 *   MAIL_ROLE_VIEW    the view ROM (make view) waits for a state, draws it,
 *                     shows it and acknowledges it. Nothing else moves Mario.
 *
 * Handshake: the writer fills s, then increments seq. The view ROM answers
 * with ack = seq once that state's picture is on screen.
 *
 * Every field is 32 bits and little endian, so the host and the ARM agree on
 * the layout. Floats travel as their bit patterns.
 */
#ifndef DEMO_MAILBOX_H
#define DEMO_MAILBOX_H

/* int is 32 bits on the ARM and on the hosts the runners are built for; on
 * the Game Boy's compiler it is 16, and long is 32. Checked below. */
#ifdef __SDCC
typedef long mb_s32;
typedef unsigned long mb_u32;
#else
typedef int mb_s32;
typedef unsigned int mb_u32;
#endif

#define MAILBOX_ADDR 0x0203FF00u
#define MAILBOX_ADDR_GB 0xC000u /* the Game Boy view ROM (gb/): the bottom of its work RAM */
#define MAILBOX_MAGIC 0x3436424Du /* "MB64" */
#define MAIL_ROLE_SOURCE 1
#define MAIL_ROLE_VIEW 2

struct MailState {
    mb_s32 level;        /* 0 Bob-omb Battlefield, 1 Whomp's Fortress, 2 Cool Cool Mountain, 3 Bowser in the Dark World */
    mb_s32 quality;      /* quality step to draw at (0 = best), or -1: the ROM's governor chooses */
    mb_u32 globalTimer; /* gGlobalTimer */
    mb_u32 action;      /* gMarioState->action */
    mb_u32 pos[3];      /* gMarioState->pos, float bits */
    mb_u32 forwardVel;  /* float bits */
    mb_u32 floorHeight; /* float bits */
    mb_s32 faceYaw;      /* gMarioState->faceAngle[1] */
    mb_u32 gfxPos[3];   /* gMarioObject->header.gfx.pos, float bits */
    mb_s32 gfxAngle[3];  /* gMarioObject->header.gfx.angle */
    mb_s32 animID;       /* gMarioObject->header.gfx.animInfo.animID, -1: none */
    mb_s32 animFrame;
    mb_s32 animYTrans;
    mb_s32 cam[3];       /* camera position, world units */
    mb_u32 camYaw, camPitch; /* binary angles, 0x10000 = 360 degrees */
    mb_u32 flags;         /* MAIL_FLAG_* */
};

#define MAIL_FLAG_NO_MARIO 1 /* draw the scene without Mario and his shadow (another console draws him) */
#define MAIL_FLAG_FACETS 2   /* draw each triangle of the level in a colour of its own (its number), so that the
                              * picture tells which pixels belong to one triangle; set for a whole run */

struct Mailbox {
    mb_u32 magic;        /* MAILBOX_MAGIC once the ROM has started */
    mb_u32 role;         /* MAIL_ROLE_* */
    mb_u32 seq;          /* incremented by whoever writes s */
    mb_u32 ack;          /* view ROM: the seq whose picture is on screen */
    mb_u32 vblanks;      /* view ROM: VBlanks from the state's arrival to its picture */
    mb_u32 renderCycles; /* view ROM: CPU cycles spent drawing it */
    mb_u32 width, height; /* view ROM: size the picture was drawn at, before the screen scales it */
    struct MailState s;
};

typedef char mailbox_state_is_25_words[sizeof(struct MailState) == 100 ? 1 : -1];
typedef char mailbox_is_33_words[sizeof(struct Mailbox) == 132 ? 1 : -1];

/* Mario's pose as the N64 handed it to its graphics chip (m64_runner --poses):
 * for each of his 20 animated parts, the matrix from the part's own
 * coordinates to view space (x right, y up, z forward). m[p][0..8]: rows for
 * the part's x, y, z axes, times 1024 (his model is drawn at a quarter size,
 * so they fit [-256, 256]); m[p][9..11]: the part's origin, world units.
 * view = (x * row0 + y * row1 + z * row2) / 1024 + origin. A console that
 * takes it finds it right after the mailbox. */
#define MAIL_POSE_PARTS 20
struct MailPose {
    mb_u32 valid;                    /* bit p: part p was drawn this frame */
    short m[MAIL_POSE_PARTS][12];
};
typedef char mailpose_is_484_bytes[sizeof(struct MailPose) == 484 ? 1 : -1];

#define MAILBOX ((volatile struct Mailbox *) MAILBOX_ADDR)

#endif
