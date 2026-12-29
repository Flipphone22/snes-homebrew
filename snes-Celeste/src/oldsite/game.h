#ifndef OLD_SITE_GAME_H
#define OLD_SITE_GAME_H

// What Celeste Old Site (Amegpo's mod of the PICO-8 game) adds to the game in
// mainBankZero.c, which includes this file when OLD_SITE is defined.
//
// The cartridge moves an object and then updates it, one object after another,
// with the dream blocks first and the player last. A game tick here starts half
// way through that: the player's update, everything else, the player's move.
// The order of events is the same.

#define COLLISION_SOLID 0x01u
#define COLLISION_DREAM 0x40u
#define COLLISION_ICE 0x80u

#define DREAM_DASH_SPEED FLOAT_TO_FIXED(3.0f)
#define DREAM_DASH_DIAGONAL_SPEED ((fixed_t)0x00021F0C) // 3 * 0.7071
#define DREAM_COLLISIONS_TO_DIE 3u

static bool OBJ_isSolidAt(struct sPlayerData *PORT_PLAYER_THIS, int16_t xOffset, int16_t yOffset);
fixed_t approachFixed(fixed_t current, fixed_t target, fixed_t amount);
static void carryPlayer(int16_t left, int16_t top, int8_t pixels);

struct sBadeline GLOBAL_Badeline;
uint8_t GLOBAL_TokenFrame;     // 0 to 3, the turn of every token
bool GLOBAL_AllTokensCollected;

// The rest of the player's state; the other consoles' tests know the layout of sPlayerData.
static struct sPlayerExtra {
    bool dreaming;
    bool jumpWasHeld;
    bool dashWasHeld;
    bool wasOnGround;
    int8_t lastDashX;
    int8_t lastDashY;
    uint8_t dashEffectTime;
    uint8_t jumpBuffer;
    uint8_t walkTime;
    uint8_t dreamCollisions; // in a row
} s_player;

static bool s_playerDied; // in this tick: the room has started again
static uint8_t s_tokensLeft;
static uint8_t s_tokenTime;

// ---------------------------------------------------------------- what the player touches

// The player's hitbox is 6 x 5, at 1, 3. True when it overlaps the box given.
static bool playerOverlaps(int16_t left, int16_t top, uint8_t width, uint8_t height)
{
    int16_t x = GLOBAL_PlayerData.objData.pos.x + 1;
    int16_t y = GLOBAL_PlayerData.objData.pos.y + 3;
    return GLOBAL_PlayerData.spawnState == PLAYER_SPAWN_DONE &&
           x + 6 > left && x < left + width && y + 5 > top && y < top + height;
}

static uint8_t flagsAt(int16_t x, int16_t y)
{
    uint8_t cell; // in two steps, or the Neo Geo Pocket's compiler gets it wrong
    if ((uint16_t)x >= 128u || (uint16_t)y >= 128u) {
        return 0;
    }
    cell = (uint8_t)(((uint8_t)y & 0xF8u) << 1);
    cell |= (uint8_t)x >> 3;
    return GLOBAL_ActiveLevel.collisionFlagsArr[cell];
}

// The collision flags of every tile a box touches, if it is no wider or taller than a tile and a pixel.
static uint8_t flagsUnder(int16_t left, int16_t top, int16_t right, int16_t bottom)
{
    return flagsAt(left, top) | flagsAt(right, top) | flagsAt(left, bottom) | flagsAt(right, bottom);
}

// Of the tiles that the player's hitbox, moved by the offsets and made bigger by "grow" on every side, touches.
static uint8_t flagsUnderPlayer(int8_t xOffset, int8_t yOffset, uint8_t grow)
{
    int16_t left = GLOBAL_PlayerData.objData.pos.x + xOffset + 1 - grow;
    int16_t top = GLOBAL_PlayerData.objData.pos.y + yOffset + 3 - grow;
    uint8_t twice = (uint8_t)(grow << 1);
    return flagsUnder(left, top, left + 5 + twice, top + 4 + twice);
}

// speed * 0.2, as the cartridge rounds it: a long multiplication by 13107 / 65536,
// from the lowest bit up, which drops what is below the point as it goes.
static fixed_t oneFifth(fixed_t speed)
{
    uint16_t factor = 13107u;
    fixed_t result = 0;
    uint8_t bit;
    for (bit = 0; bit < 16u; bit++) {
        if ((factor & 1u) != 0u) {
            result += speed;
        }
        result >>= 1;
        factor >>= 1;
    }
    return result;
}

static fixed_t inDirection(int8_t direction, fixed_t speed)
{
    if (direction == 0) {
        return 0;
    }
    return (direction > 0) ? speed : -speed;
}

static uint8_t dashesAllowed(void)
{
    return GLOBAL_PlayerData.doubleDashUnlocked ? 2u : 1u;
}

// When there is no room for another object, one that matters takes the place of some smoke.
static void freeObjectSlot(void)
{
    uint8_t smoke = 0;
    uint8_t i;
    for (i = 1; i < GLOBAL_OBJ_LIST_SIZE; i++) {
        if (GLOBAL_OBJList[i].eType == OBJ_UNUSED) {
            return;
        }
        if (GLOBAL_OBJList[i].eType == OBJ_SMOKE) {
            smoke = i;
        }
    }
    if (smoke != 0u) {
        GLOBAL_OBJList[smoke].eType = OBJ_UNUSED;
    }
}

// ---------------------------------------------------------------- dream blocks

// The cartridge joins the tiles of dream blocks into rectangles. Each one makes the
// same test and has the same effect, and together they cover exactly those tiles
// (python/oldSite.py checks this), so the tiles' collision flag does for all of them.

// dream_block_at. The right and bottom edges belong to a block too, so the
// smallest step back from the point may be in one.
static bool isDreamBlockAt(fixed_t x, fixed_t y)
{
    return (flagsUnder((int16_t)((x - 1) >> 16), (int16_t)((y - 1) >> 16),
                       (int16_t)(x >> 16), (int16_t)(y >> 16)) & COLLISION_DREAM) != 0u;
}

static void dreamBlocksUpdate(void)
{
    struct sPlayerData *player = &GLOBAL_PlayerData;
    fixed_t left, right, top, bottom, speed;

    if (s_player.dashEffectTime <= 2u || (flagsUnderPlayer(0, 0, 1u) & COLLISION_DREAM) == 0u) {
        return;
    }
    // Where the dash is about to take the player.
    left = INT_TO_FIXED(player->objData.pos.x + 2) + player->spd.x;
    right = left + INT_TO_FIXED(4);
    top = INT_TO_FIXED(player->objData.pos.y + 1) + player->spd.y;
    bottom = top + INT_TO_FIXED(6);
    if (!isDreamBlockAt(left, top) && !isDreamBlockAt(right, bottom) &&
        !isDreamBlockAt(right, top) && !isDreamBlockAt(left, bottom)) {
        return;
    }
    speed = (s_player.lastDashX != 0 && s_player.lastDashY != 0) ? DREAM_DASH_DIAGONAL_SPEED : DREAM_DASH_SPEED;
    player->spd.x = inDirection(s_player.lastDashX, speed);
    player->spd.y = inDirection(s_player.lastDashY, speed);
    s_player.dashEffectTime = 10u;
    player->dashCounter = 2;
    player->dashesLeft = dashesAllowed();
    s_player.dreaming = true;
}

// ---------------------------------------------------------------- the flying strawberry

// It hovers, and flies away when the player dashes. Returns false once it is gone.
static bool flyingBerryMove(OBJ_DATA *berry)
{
    // The hovering speed in each tick, half a pixel at most: up, and then down.
    static const uint16_t speeds[10] = {10126, 19260, 26510, 31164, 32768, 31164, 26510, 19260, 10126, 0};
    int16_t pixels;

    berry->data.flyingBerry.remY += berry->data.flyingBerry.speedY;
    pixels = (int16_t)((berry->data.flyingBerry.remY + 0x8000L) >> 16);
    berry->data.flyingBerry.remY -= INT_TO_FIXED(pixels);
    berry->pos.y += pixels;

    if (berry->data.flyingBerry.isFlying) {
        if (berry->data.flyingBerry.sfxDelay != 0u) {
            berry->data.flyingBerry.sfxDelay--;
            if (berry->data.flyingBerry.sfxDelay == 0u) {
                playSoundEffect(SOUND_EFFECT_FLYING_BERRY);
            }
        }
        berry->data.flyingBerry.speedY = approachFixed(berry->data.flyingBerry.speedY, FLOAT_TO_FIXED(-3.5f), FLOAT_TO_FIXED(0.25f));
        return berry->pos.y >= -16;
    }
    berry->data.flyingBerry.isFlying = GLOBAL_PlayerData.hasDashed;
    berry->data.flyingBerry.speedY = (berry->data.flyingBerry.frameCount < 10u) ?
        (fixed_t)speeds[berry->data.flyingBerry.frameCount] : -(fixed_t)speeds[berry->data.flyingBerry.frameCount - 10u];
    berry->data.flyingBerry.frameCount++;
    if (berry->data.flyingBerry.frameCount == 20u) {
        berry->data.flyingBerry.frameCount = 0;
    }
    return true;
}

// ---------------------------------------------------------------- Badeline

// She does what the player did 30 updates ago. Three bytes hold one update: the place
// (x is -7 to 127 and y is -10 to 134, always whole), and the sprite, its direction
// and the smoke the player made.
#define HISTORY_LENGTH 30u
#define HISTORY_X_OFFSET 8
#define HISTORY_Y_OFFSET 16
#define HISTORY_SPRITE 0x07u
#define HISTORY_FLIPPED 0x08u
#define HISTORY_SMOKE 0x10u       // where the player is
#define HISTORY_SMOKE_FEET 0x20u
#define HISTORY_SMOKE_LEFT 0x40u  // against a wall
#define HISTORY_SMOKE_RIGHT 0x80u

#define BADELINE_FIRST_ROOM 16u
#define BADELINE_LAST_ROOM 29u
#define BADELINE_ROOM_WITHOUT 22u // the one with the big chest
#define BADELINE_APPEARS 30u
#define BADELINE_HAIR_APPEARS 33u
#define BADELINE_KILLS 70u

// The Neo Geo Pocket's compiler reserves too little for an array of a struct without a name.
struct sHistory {
    uint8_t x;
    uint8_t y;
    uint8_t look;
};
static struct sHistory s_history[HISTORY_LENGTH];
static uint8_t s_historyNext; // the oldest, once there are 30
static uint8_t s_smokeMade;   // HISTORY_SMOKE flags since the last update

static void makeSmoke(uint8_t where)
{
    int16_t x = GLOBAL_PlayerData.objData.pos.x;
    int16_t y = GLOBAL_PlayerData.objData.pos.y;
    if (where == HISTORY_SMOKE_FEET) y += 4;
    if (where == HISTORY_SMOKE_LEFT) x -= 6;
    if (where == HISTORY_SMOKE_RIGHT) x += 6;
    s_smokeMade |= where;
    initObject(OBJ_SMOKE, x, y);
}

static void rememberPlayer(uint8_t sprite)
{
    s_history[s_historyNext].x = (uint8_t)(GLOBAL_PlayerData.objData.pos.x + HISTORY_X_OFFSET);
    s_history[s_historyNext].y = (uint8_t)(GLOBAL_PlayerData.objData.pos.y + HISTORY_Y_OFFSET);
    s_history[s_historyNext].look = sprite | (GLOBAL_PlayerData.isFliped ? HISTORY_FLIPPED : 0u) | s_smokeMade;
    s_smokeMade = 0;
    s_historyNext++;
    if (s_historyNext == HISTORY_LENGTH) {
        s_historyNext = 0;
    }
}

static void badelineInit(void)
{
    uint8_t room = (uint8_t)GLOBAL_ActiveLevel.currentRoomID;
    uint8_t i;
    GLOBAL_Badeline.isHere = room >= BADELINE_FIRST_ROOM && room <= BADELINE_LAST_ROOM && room != BADELINE_ROOM_WITHOUT;
    GLOBAL_Badeline.isVisible = false;
    GLOBAL_Badeline.hasHair = false;
    GLOBAL_Badeline.timer = 1; // the tick that makes the room counts
    s_historyNext = 0;
    s_smokeMade = 0;
    for (i = 0; i < HISTORY_LENGTH; i++) {
        s_history[i].look = 0; // no smoke
    }
}

// Returns true when she has caught the player.
static bool badelineUpdate(void)
{
    struct sBadeline *badeline = &GLOBAL_Badeline;
    uint8_t look = s_history[s_historyNext].look;

    if (!badeline->isHere) {
        return false;
    }
    if (badeline->timer <= BADELINE_KILLS) {
        badeline->timer++;
    }
    if (badeline->timer <= BADELINE_APPEARS) {
        return false;
    }
    badeline->x = (int16_t)s_history[s_historyNext].x - HISTORY_X_OFFSET;
    badeline->y = (int16_t)s_history[s_historyNext].y - HISTORY_Y_OFFSET;
    badeline->sprite = look & HISTORY_SPRITE;
    badeline->isFlipped = (look & HISTORY_FLIPPED) != 0u;
    badeline->isVisible = true;
    badeline->hasHair = badeline->timer >= BADELINE_HAIR_APPEARS;
    if ((look & HISTORY_SMOKE) != 0u) initObject(OBJ_SMOKE, badeline->x, badeline->y);
    if ((look & HISTORY_SMOKE_FEET) != 0u) initObject(OBJ_SMOKE, badeline->x, badeline->y + 4);
    if ((look & HISTORY_SMOKE_LEFT) != 0u) initObject(OBJ_SMOKE, badeline->x - 6, badeline->y);
    if ((look & HISTORY_SMOKE_RIGHT) != 0u) initObject(OBJ_SMOKE, badeline->x + 6, badeline->y);
    return badeline->timer > BADELINE_KILLS && playerOverlaps(badeline->x, badeline->y, 8u, 8u);
}

// ---------------------------------------------------------------- tokens

static void tokenInit(uint8_t index)
{
    GLOBAL_OBJList[index].data.token.isCollected = false;
    s_tokensLeft++;
    GLOBAL_AllTokensCollected = false;
}

static void tokenUpdate(uint8_t index)
{
    OBJ_DATA *token = &GLOBAL_OBJList[index];
    uint8_t i;

    if (token->data.token.isCollected || !playerOverlaps(token->pos.x, token->pos.y, 8u, 8u)) {
        return;
    }
    token->data.token.isCollected = true;
    initObject(OBJ_SMOKE, token->pos.x, token->pos.y);
    playSoundEffect(SOUND_EFFECT_TOKEN);
    s_tokensLeft--;
    if (s_tokensLeft == 0u) {
        GLOBAL_AllTokensCollected = true;
        for (i = 1; i < GLOBAL_OBJ_LIST_SIZE; i++) {
            if (GLOBAL_OBJList[i].eType == OBJ_TOKEN) {
                initObject(OBJ_SMOKE, GLOBAL_OBJList[i].pos.x, GLOBAL_OBJList[i].pos.y);
            }
        }
    }
}

static void turnTokens(void)
{
    s_tokenTime++;
    if (s_tokenTime == 5u) {
        s_tokenTime = 0;
        GLOBAL_TokenFrame = (GLOBAL_TokenFrame + 1u) & 3u;
    }
}

// ---------------------------------------------------------------- a room

// Before a room's objects are made.
static void oldSiteRoomInit(void)
{
    static const struct sPlayerExtra newPlayer = {0};
    s_player = newPlayer;
    s_tokensLeft = 0;
    s_tokenTime = 0;
    GLOBAL_TokenFrame = 0;
    GLOBAL_AllTokensCollected = true;
    GLOBAL_PausePlayerFrames = 0;
    badelineInit();
}

#endif // OLD_SITE_GAME_H
