#ifndef OLD_SITE_PLAYER_H
#define OLD_SITE_PLAYER_H

// The player of Old Site: the cartridge's own numbers and order of events, because
// dream blocks throw the player out at a speed that depends on both.

#define RUN_SPEED INT_TO_FIXED(1)
#define RUN_ACCEL ((fixed_t)0x00009999)       // 0.6
#define RUN_ACCEL_AIR ((fixed_t)0x00006666)   // 0.4
#define RUN_ACCEL_ICE ((fixed_t)0x00000CCC)   // 0.05
#define RUN_DECCEL ((fixed_t)0x00002666)      // 0.15
#define FALL_SPEED INT_TO_FIXED(2)
#define FALL_SPEED_WALL ((fixed_t)0x00006666) // 0.4
#define HANG_SPEED ((fixed_t)0x00002666)      // 0.15: half the gravity below this
#define JUMP_SPEED INT_TO_FIXED(-2)
#define DASH_SPEED INT_TO_FIXED(5)
#define DASH_SPEED_DIAGONAL ((fixed_t)0x00038914) // 5 * 0.7071
#define DASH_TARGET INT_TO_FIXED(2)
#define DASH_TARGET_UP ((fixed_t)0xFFFE8000)      // -2 * 0.75
#define DASH_ACCEL ((fixed_t)0x00018000)          // 1.5
#define DASH_ACCEL_DIAGONAL ((fixed_t)0x00010F86) // 1.5 * 0.7071

#define SPAWN_SPRITE_JUMPING 3u // as numbered on the PICO-8
#define SPAWN_SPRITE_LANDED 6u

static void startDash(struct sPlayerData *player, int8_t inputX, int8_t inputY)
{
    int8_t x = inputX;

    makeSmoke(HISTORY_SMOKE);
    player->dashesLeft--;
    player->dashCounter = 4;
    player->hasDashed = true;
    s_player.dashEffectTime = 10u;
    if (inputX != 0 && inputY != 0) {
        player->spd.x = inDirection(inputX, DASH_SPEED_DIAGONAL);
        player->spd.y = inDirection(inputY, DASH_SPEED_DIAGONAL);
    } else if (inputX != 0 || inputY != 0) {
        player->spd.x = inDirection(inputX, DASH_SPEED);
        player->spd.y = inDirection(inputY, DASH_SPEED);
    } else {
        x = player->isFliped ? -1 : 1;
        player->spd.x = INT_TO_FIXED(x);
        player->spd.y = 0;
    }
    s_player.lastDashX = x;
    s_player.lastDashY = inputY;
    playSoundEffect(SOUND_EFFECT_DASH_START);
    GLOBAL_FreezeFrames = 2;
    GLOBAL_ActiveLevel.shakeFrames = 6;
    player->dashTarget.x = inDirection(x, DASH_TARGET);
    player->dashTarget.y = (inputY < 0) ? DASH_TARGET_UP : inDirection(inputY, DASH_TARGET);
    player->dashAccel.x = (inputY != 0) ? DASH_ACCEL_DIAGONAL : DASH_ACCEL;
    player->dashAccel.y = (x != 0) ? DASH_ACCEL_DIAGONAL : DASH_ACCEL;
}

static void jump(struct sPlayerData *player)
{
    int8_t wall;

    if (player->graceTimer > 0u) {
        playSoundEffect(SOUND_EFFECT_JUMP);
        s_player.jumpBuffer = 0;
        player->graceTimer = 0;
        player->spd.y = JUMP_SPEED;
        makeSmoke(HISTORY_SMOKE_FEET);
        return;
    }
    wall = OBJ_isSolidAt(player, -3, 0) ? -1 : OBJ_isSolidAt(player, 3, 0) ? 1 : 0;
    if (wall != 0) {
        playSoundEffect(SOUND_EFFECT_WALL_JUMP);
        s_player.jumpBuffer = 0;
        player->spd.y = JUMP_SPEED;
        player->spd.x = inDirection(-wall, RUN_SPEED + INT_TO_FIXED(1));
        if ((flagsUnderPlayer((int8_t)(wall * 3), 0, 0) & COLLISION_ICE) == 0u) {
            makeSmoke((wall < 0) ? HISTORY_SMOKE_LEFT : HISTORY_SMOKE_RIGHT);
        }
    }
}

static void runAndFall(struct sPlayerData *player, int8_t inputX, bool onGround)
{
    fixed_t accel = RUN_ACCEL;
    fixed_t fallSpeed = FALL_SPEED;
    fixed_t gravity = FP_GRAVITY;

    // Not with "? :", in which the Neo Geo Pocket's compiler makes 0.6 negative.
    if (!onGround) {
        accel = RUN_ACCEL_AIR;
    } else if ((flagsUnderPlayer(0, 1, 0) & COLLISION_ICE) != 0u) {
        accel = RUN_ACCEL_ICE;
    }
    if (FIXED_ABS(player->spd.x) > RUN_SPEED) {
        player->spd.x = approachFixed(player->spd.x, (player->spd.x > 0) ? RUN_SPEED : -RUN_SPEED, RUN_DECCEL);
    } else {
        player->spd.x = approachFixed(player->spd.x, inDirection(inputX, RUN_SPEED), accel);
    }
    if (player->spd.x != 0) {
        player->isFliped = (player->spd.x < 0);
    }

    if (FIXED_ABS(player->spd.y) <= HANG_SPEED) {
        gravity = FIXED_MUL_HALF(gravity);
    }
    if (inputX != 0 && OBJ_isSolidAt(player, inputX, 0) && (flagsUnderPlayer(inputX, 0, 0) & COLLISION_ICE) == 0u) {
        fallSpeed = FALL_SPEED_WALL;
        if (randint16(0, 9) < 2) {
            makeSmoke((inputX < 0) ? HISTORY_SMOKE_LEFT : HISTORY_SMOKE_RIGHT);
        }
    }
    if (!onGround) {
        player->spd.y = approachFixed(player->spd.y, fallSpeed, gravity);
    }
}

static uint8_t playerSprite(int8_t inputX, bool onGround)
{
    static const uint8_t walk[4] = {PLAYER_SPRITE_IDLE, PLAYER_SPRITE_WALK_1, PLAYER_SPRITE_WALK_2, PLAYER_SPRITE_WALK_3};

    if (!onGround) {
        return OBJ_isSolidAt(&GLOBAL_PlayerData, inputX, 0) ? PLAYER_SPRITE_WALL : PLAYER_SPRITE_WALK_2;
    }
    if ((GLOBAL_InputState & PORT_INPUT_DOWN_MASK) != 0u) {
        return PLAYER_SPRITE_DOWN;
    }
    if ((GLOBAL_InputState & PORT_INPUT_UP_MASK) != 0u) {
        return PLAYER_SPRITE_UP;
    }
    if (GLOBAL_PlayerData.spd.x == 0 || (GLOBAL_InputState & (PORT_INPUT_LEFT_MASK | PORT_INPUT_RIGHT_MASK)) == 0u) {
        return PLAYER_SPRITE_IDLE;
    }
    return walk[(s_player.walkTime >> 2) & 3u];
}

// The number on the PICO-8 of one of the player's sprites.
static uint8_t playerSpriteNumber(uint8_t sprite)
{
    switch (sprite) {
        case PLAYER_SPRITE_WALK_1: return 2u;
        case PLAYER_SPRITE_WALK_2: return 3u;
        case PLAYER_SPRITE_WALK_3: return 4u;
        case PLAYER_SPRITE_WALL: return 5u;
        case PLAYER_SPRITE_DOWN: return 6u;
        case PLAYER_SPRITE_UP: return 7u;
        default: return 1u;
    }
}

static void playerDie(void)
{
    int16_t x = GLOBAL_PlayerData.objData.pos.x + 4;
    int16_t y = GLOBAL_PlayerData.objData.pos.y + 4;

    playSoundEffect(SOUND_EFFECT_DEATH);
    GLOBAL_DeathCount++;
    playerInit(&GLOBAL_PlayerData);
    GLOBAL_ActiveLevel.shakeFrames = 10;
    port_spawnDeadParticles(x, y);
    port_restoreRoomRuntimeObjectsForSpriteRebuild();
    updateAllObjects();
    s_playerDied = true;
}

// The cartridge's player.update.
static void playerUpdateAlive(struct sPlayerData *player)
{
    bool jumpHeld = (GLOBAL_InputState & PORT_INPUT_B_MASK) != 0u;
    bool dashHeld = (GLOBAL_InputState & PORT_INPUT_Y_MASK) != 0u;
    bool dashPressed;
    bool onGround;
    int8_t inputX = 0;
    int8_t inputY = 0;
    uint8_t sprite;

    if (GLOBAL_PausePlayerFrames != 0u) { // while the big chest opens
        GLOBAL_PausePlayerFrames--;
        return;
    }
    if ((GLOBAL_InputState & PORT_INPUT_RIGHT_MASK) != 0u) {
        inputX = 1;
    } else if ((GLOBAL_InputState & PORT_INPUT_LEFT_MASK) != 0u) {
        inputX = -1;
    }
    if ((GLOBAL_InputState & PORT_INPUT_UP_MASK) != 0u) {
        inputY = -1;
    } else if ((GLOBAL_InputState & PORT_INPUT_DOWN_MASK) != 0u) {
        inputY = 1;
    }

    if (OBJ_isDeathAt(player, 0, 0)) {
        playerDie();
        return;
    }

    if (s_player.dreaming && (flagsUnderPlayer(0, 0, 0) & COLLISION_DREAM) == 0u) { // out of a dream block
        s_player.dreaming = false;
        s_player.dashEffectTime = 0;
        player->dashCounter = 0;
        player->dashesLeft = dashesAllowed();
        if (jumpHeld && !isDreamBlockAt(INT_TO_FIXED(player->objData.pos.x + 4), INT_TO_FIXED(player->objData.pos.y - 4))) {
            player->spd.y = JUMP_SPEED;
        }
    }

    if (player->objData.pos.y > 128 || s_player.dreamCollisions >= DREAM_COLLISIONS_TO_DIE) {
        playerDie();
        return;
    }

    onGround = OBJ_isSolidAt(player, 0, 1);
    if (onGround && !s_player.wasOnGround) {
        makeSmoke(HISTORY_SMOKE_FEET);
    }
    s_player.wasOnGround = onGround;

    if (jumpHeld && !s_player.jumpWasHeld) {
        s_player.jumpBuffer = 4u;
    } else if (s_player.jumpBuffer != 0u) {
        s_player.jumpBuffer--;
    }
    s_player.jumpWasHeld = jumpHeld;
    dashPressed = dashHeld && !s_player.dashWasHeld;
    s_player.dashWasHeld = dashHeld;

    if (onGround) {
        player->graceTimer = 6u;
        if (player->dashesLeft < dashesAllowed()) {
            playSoundEffect(SOUND_EFFECT_DASH_RESTORED);
            player->dashesLeft = dashesAllowed();
        }
    } else if (player->graceTimer != 0u) {
        player->graceTimer--;
    }

    if (s_player.dashEffectTime != 0u) {
        s_player.dashEffectTime--;
    }
    if (player->dashCounter > 0) {
        makeSmoke(HISTORY_SMOKE);
        player->dashCounter--;
        player->spd.x = approachFixed(player->spd.x, player->dashTarget.x, player->dashAccel.x);
        player->spd.y = approachFixed(player->spd.y, player->dashTarget.y, player->dashAccel.y);
    } else {
        runAndFall(player, inputX, onGround);
        if (s_player.jumpBuffer != 0u) {
            jump(player);
        }
        if (dashPressed) {
            if (player->dashesLeft != 0u) {
                startDash(player, inputX, inputY);
            } else {
                playSoundEffect(SOUND_EFFECT_DASH_MISFIRE);
                makeSmoke(HISTORY_SMOKE);
            }
        }
    }

    s_player.walkTime++;
    sprite = playerSprite(inputX, onGround);
    player->eSriteState = (enum ePlayerSprite)sprite;
    player->objData.oamTile = sprite;
    player->objData.oamProps = PORT_PLAYER_OAM_PROPS(player, s_player.dashEffectTime);
    player->objData.flags |= OBJ_FLAG_DIRTY;

    if (player->objData.pos.y < -4 && GLOBAL_ActiveLevel.currentRoomID < ROOM_TITLE_SUMMIT_ROOM) {
        if (GLOBAL_AllTokensCollected) {
            LoadNextRoom();
            return;
        }
        player->objData.pos.y = -4;
        player->spd.y = 0;
    }

    rememberPlayer(playerSpriteNumber(sprite));

    // The cartridge does this as it draws the player.
    if (player->objData.pos.x < -1 || player->objData.pos.x > 121) {
        player->objData.pos.x = FIXED_CLAMP(player->objData.pos.x, -1, 121);
        player->spd.x = 0;
    }
}

PORT_FUNC_NES6_SNES1
#if defined(__clang__)
__attribute__((noinline)) // the linker scripts place it by its name
#endif
void playerUpdate(struct sPlayerData *PORT_PLAYER_THIS)
{
    struct sPlayerData *player = &GLOBAL_PlayerData;

    if (player->spawnState != PLAYER_SPAWN_DONE) {
        playerSpawnUpdate(player);
        if (player->spawnState != PLAYER_SPAWN_DONE) {
            return;
        }
        player->posF.x = 0;
        player->posF.y = 0;
    }
    playerUpdateAlive(player);
}

// ---------------------------------------------------------------- the move

// Whole pixels to move, rounded; the rest is kept for the next tick.
static int8_t pixelsToMove(fixed_t *rest, fixed_t speed)
{
    // In small steps: the Neo Geo Pocket's compiler adds wrongly to a long that a pointer leads to.
    fixed_t moved = *rest;
    int16_t pixels;
    moved += speed;
    pixels = (int16_t)((moved + 0x8000L) >> 16);
    *rest = moved - INT_TO_FIXED(pixels);
    return (int8_t)pixels;
}

// The cartridge's loops take one step more than asked, so the player always stops
// against a wall. Not moving is a step too: in a dream block it can be a collision.
static bool moveX(struct sPlayerData *player, int8_t pixels)
{
    int8_t step = (pixels > 0) ? 1 : (pixels < 0) ? -1 : 0;
    uint8_t steps = (uint8_t)((pixels < 0) ? -pixels : pixels) + 1u;

    if (step == 0 && !s_player.dreaming) {
        return false;
    }
    for (; steps != 0u; steps--) {
        if (OBJ_isSolidAt(player, step, 0)) {
            player->spd.x = 0;
            player->posF.x = 0;
            return true;
        }
        player->objData.pos.x += step;
    }
    return false;
}

static bool moveY(struct sPlayerData *player, int8_t pixels)
{
    int8_t step = (pixels > 0) ? 1 : (pixels < 0) ? -1 : 0;
    uint8_t steps = (uint8_t)((pixels < 0) ? -pixels : pixels) + 1u;

    if (step == 0 && !s_player.dreaming) {
        return false;
    }
    for (; steps != 0u; steps--) {
        if (OBJ_isSolidAt(player, 0, step)) {
            player->spd.y = 0;
            player->posF.y = 0;
            return true;
        }
        player->objData.pos.y += step;
    }
    return false;
}

// From a platform, when it has moved: takes the player on top of it along.
static void carryPlayer(int16_t left, int16_t top, int8_t pixels)
{
    if (pixels != 0 && !playerOverlaps(left, top, 16u, 8u) && playerOverlaps(left, top - 1, 16u, 8u)) {
        if (OBJ_isSolidAt(&GLOBAL_PlayerData, pixels, 0)) {
            GLOBAL_PlayerData.spd.x = 0;
            GLOBAL_PlayerData.posF.x = 0;
        } else {
            GLOBAL_PlayerData.objData.pos.x += pixels;
        }
    }
}

static void playerMove(void)
{
    struct sPlayerData *player = &GLOBAL_PlayerData;
    uint8_t collisions = 0;

    if (player->spawnState != PLAYER_SPAWN_DONE) {
        return; // playerSpawnUpdate moves the player
    }
    if (moveX(player, pixelsToMove(&player->posF.x, player->spd.x))) collisions++;
    if (moveY(player, pixelsToMove(&player->posF.y, player->spd.y))) collisions++;
    if (collisions == 0u) {
        s_player.dreamCollisions = 0;
    } else if (s_player.dreaming) {
        s_player.dreamCollisions += collisions;
    }
}

// Everything but the player.
static void updateRoom(void)
{
    if (s_playerDied) {
        s_playerDied = false;
        return;
    }
    dreamBlocksUpdate();
    if (badelineUpdate()) {
        playerDie();
        s_playerDied = false;
        return;
    }
    updateAllObjects();
    turnTokens();
}

#endif // OLD_SITE_PLAYER_H
